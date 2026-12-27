#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSUIGroupInfo.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcGroupNameDialog.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

class cIGZBuffer;
class cIGZLegacyImage;
class cIGZWinBtn;
class cIGZWinText;
class cITSInventory;
class cITSNeighbor;
class cITSNeighborhood;
class cITSPerson;
class cITSWinListBox;

namespace ifaces {
class cIGZWin;
class cITSFamilyManager;
class cITSNeighborManager;
class GscObjectTable;
} // namespace ifaces

// The Manage Groups dialog's own face (iid 0x4f8f6fa9, 4 slots).
class cITSWinProcManageGroups : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x4f8f6fa9;
    virtual bool Show() = 0; // slot 3
};

// cTSWinProcManageGroups (0x11c bytes; RVAs 1.18.0.187): the dialog in which a Sim's groups of friends are made, named,
// filled and deleted; the player calls a whole group over with them.
//   +0x00 cRZWinProc4 (game vtable 0xdeec20, 35 slots)
//   +0x08 cITSWinProcManageGroups (0xdeecb0, 4 slots)
//   +0x0c cITSObjectDialog (0xdeecc4, 13 slots)
//
// The neighbourhood keeps the groups as inventory tokens (id, the name's index in the string table, the members); the
// dialog works on its own copies and writes the changed ones back when the player accepts. Of all groups it shows those
// the caller, the Sim the dialog was opened for, belongs to. cTSWinProcPhoneGroupDialog derives from it.
class cTSWinProcManageGroups : public cRZWinProc4, public cITSWinProcManageGroups, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x11c;
    static constexpr uint32_t kOriginalVTable = 0xdeec20;
    static constexpr uint32_t kOriginalFaceVTable = 0xdeecb0;
    static constexpr uint32_t kOriginalObjectVTable = 0xdeecc4;

    static constexpr uint32_t kScriptInstance = 0xcafe0050;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandRowSelected = 0x1949781a; // param2 the list box

    // The controls of the script.
    static constexpr uint32_t kRemoveButton = 0x1000;
    static constexpr uint32_t kAddButton = 0x2000;
    static constexpr uint32_t kNeighborList = 0x5000;
    static constexpr uint32_t kMemberList = 0x6000;
    static constexpr uint32_t kGroupList = 0x7000;
    static constexpr uint32_t kPortraitFrame = 0x9000;
    static constexpr uint32_t kAcceptButton = 0xaaaa;
    static constexpr uint32_t kCancelButton = 0xbbbb;
    static constexpr uint32_t kCapacityText = 0xc000;
    static constexpr uint32_t kProperties = 0xcccc;
    static constexpr uint32_t kNeighborsHeading = 0xd001;
    static constexpr uint32_t kGroupsHeading = 0xd002;
    static constexpr uint32_t kTitle = 0xd003;
    static constexpr uint32_t kNewGroupButton = 0xf001;
    static constexpr uint32_t kDeleteGroupButton = 0xf002;

    // The inventory token of a group, and its properties: the members' ids follow the count, low word first.
    static constexpr uint32_t kGroupToken = 0xafe3c527;
    static constexpr int16_t kTokenVersion = 14;
    enum TokenProperty : int16_t { kVersion = 0, kGroupId = 1, kNameIndex = 2, kMemberCount = 3, kFirstMember = 4 };

    using GroupRef = cRZAutoRefCount<cTSUIGroupInfo>;
    using NeighborRef = cRZAutoRefCount<cTSUIGroupNeighborInfo>;
    using TokenRef = cRZAutoRefCount<cITSInventoryToken>;
    struct NameLess {
        bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
    };
    using TokensByName = std::map<cRZString, TokenRef, NameLess>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectVTable();

    cTSWinProcManageGroups();                    // 0x6e6742
    ~cTSWinProcManageGroups() noexcept override; // 0x6e6a53 (deleting destructor 0x6e6ca4)
    cTSWinProcManageGroups(const cTSWinProcManageGroups &) = delete;
    cTSWinProcManageGroups &operator=(const cTSWinProcManageGroups &) = delete;

    static cITSWinProcManageGroups *__cdecl Create(); // 0x6e7990: a new one's own face, not counted

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6e9079
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6e7960
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6e9ef2: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6ea765: lets go of it all
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x6ea56b
    bool OnTick(ifaces::cIGZWin *window) override; // slot 24, 0x6ea855: asks for the first group's name, once

    // Slot 25 does nothing and answers false, here (folded 0x18a7a0) and in cTSWinProcPhoneGroupDialog.
    virtual bool UnidentifiedSlot25(uint32_t) { return false; }
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 26, 0x6ea507
    virtual cITSObjectDialog *AsObjectDialog() { return this; }                  // slot 27 (folded 0x6e70ed)
    virtual uint32_t GetCaller() { return mCaller; }                             // slot 28 (folded 0x2309ea)
    virtual bool AcceptGroups();                         // slot 29, 0x6e8aa3: saves them and closes with 1
    virtual bool CancelGroups();                         // slot 30, 0x6e84cb: closes with 0
    virtual void SaveGroups();                           // slot 31, 0x6e9100: the changed ones, to the neighbourhood
    virtual void SetUpMemberList();                      // slot 32, 0x6e7cec: its columns and order
    virtual bool AddMemberRow(uint32_t personDataId);    // slot 33, 0x6e6db7
    virtual void UpdateCapacityText();                   // slot 34, 0x6e9cce: how many members a group can have

    // cITSWinProcManageGroups (+8) and cITSObjectDialog (+0xc)
    bool Show() override; // slots 3 and 8, 0x6e9886: runs the dialog modally

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x6e9568: the caller
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6e9607: the capacity text
    uint32_t GetState() override { return mState; }                       // slot 7 (folded)
    void Accept() override;                                               // slot 9, 0x6e6cc6: cancels
    void MarkClosed() override { mState = kClosed; }                      // slot 10 (folded 0x6e90f5)
    cRZString &GetName() override;                                        // slot 11, 0x6e7ae5: an empty static
    cTSObject *GetTarget() override { return mTarget; }                   // slot 12 (folded)

    // The name dialog's answers.
    void OnGroupNamed(const cIGZString *name); // 0x6e87b3: a new group of that name with the caller in it
    void OnNamingCancelled();                  // 0x6e879a

    // The window.
    bool LoadWindow();                                          // 0x6e7d84: from the script, unless there is one
    bool CloseWindow();                                         // 0x6e900c
    bool SetUpListBox(uint32_t id, uint32_t iid, void **out);   // 0x6e79d6
    bool Refill();                                              // 0x6e901e: everything from the neighbourhood
    bool UpdateTitle();                                         // 0x6e85af: the group's name, or the caller's
    void UpdateLists(bool groupsToo);                           // 0x6e9d6f
    void UpdateButtons();                                       // 0x6e9a0c
    void FillNeighborList();                                    // 0x6e71f2: the candidates outside the group
    void FillMemberList();                                      // 0x6e73be
    void FillGroupList();                                       // 0x6e7249: the caller's groups
    bool AddNeighborRow(uint32_t personDataId);                 // 0x6e6cdd
    void SelectNeighbor(uint32_t personDataId, bool candidate); // 0x6e9ae9: and shows the portrait
    void SelectFirstMember();                                   // 0x6e951e: or else the first candidate
    void SelectFirstNeighbor();                                 // 0x6e94db: or else the first member
    int32_t GetGroupRowCount();                                 // 0x6e82ec

    // The groups.
    bool AddMember();                                               // 0x6e82fb: the selected neighbour to the group
    bool RemoveMember();                                            // 0x6e8c42: the selected one from the group
    bool AskGroupName();                                            // 0x6e84fb
    bool AskDeleteGroup();                                          // 0x6e8ae7
    bool DeleteGroup();                                             // 0x6e786b: without asking
    void PickCallersGroup();                                        // 0x6e948a: the first one the caller is in
    cTSUIGroupInfo *FindGroupById(int32_t id);                      // 0x6e7c08
    cTSUIGroupInfo *FindGroupByName(const cIGZString &name);        // 0x6e7c37
    cTSUIGroupNeighborInfo *FindNeighbor(uint32_t personDataId);    // folded 0x6e7c75
    uint32_t CountPlayable(cTSUIGroupInfo *group);                  // 0x6e7c97: its members the player can play
    bool HasSavedGroup(const cIGZString &name);                     // 0x6e70f7
    void ClearGroups();                                             // 0x6e7141

    // The neighbourhood's data.
    void ReserveIds();                                 // 0x6e7d37: what the first new group's id would be
    void CommitIds();                                  // 0x6e9460: the ids given out are used up
    int16_t FindFreeString(int16_t from, int16_t end); // 0x6e7b6d: an index without a text; 0 for none
    void LoadGroups();                                 // 0x6e7ff0
    void LoadNeighbors();                              // 0x6e7414
    using FamilyIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;
    // 0x6e6eaa: takes the neighbour in, if they can be listed.
    bool AddNeighbor(uint32_t personDataId, ifaces::cITSNeighborManager *neighbors, ifaces::GscObjectTable *objects,
                     cITSNeighborhood *neighborhood, ifaces::cITSFamilyManager *families, const FamilyIds *familyIds,
                     bool candidate);
    // 0x6e7e6d: a child or older Sim in use, told by the person when there is one.
    static bool __stdcall CanBeListed(cITSNeighbor *neighbor, cITSPerson *person);

    // The lists' orders (cITSWinListBox::SortCompareFn; the cells' data is the dialog).
    static int8_t __cdecl CompareGroups(uint32_t cellDataA, uint32_t cellDataB, uint32_t idA, uint32_t idB,
                                        bool ascending); // 0x6e7f46: by name
    static int8_t __cdecl CompareNeighbors(uint32_t cellDataA, uint32_t cellDataB, uint32_t idA, uint32_t idB,
                                           bool ascending); // 0x6e7f85: the caller first, then by name

    // Unused: only the constructor (0x6e6742) and the destructor (0x6e6a53) touch +0x9c.
    struct Unidentified9C {
        uint8_t mBytes[0x2c];
    };

    uint32_t mScriptInstance = kScriptInstance;                // +0x10
    GroupRef mGroup;                                           // +0x14: the one shown
    cRZAutoRefCount<cITSWinListBox> mMemberList;               // +0x18
    cRZAutoRefCount<cIGZBuffer> mPlayableIcon;                 // +0x1c
    cRZAutoRefCount<cIGZWinText> mCapacityText;                // +0x20
    uint32_t mTextColors[4] = {kBlack, kBlack, kBlack, kBlack}; // +0x24: normal, selected, highlighted, disabled
    bool mCanSelect = true;                                    // +0x34
    cTSObject *mTarget = nullptr;                              // +0x38: the caller, not counted
    cRZAutoRefCount<cITSWinListBox> mNeighborList;             // +0x3c
    cRZAutoRefCount<cITSWinListBox> mGroupList;                // +0x40
    cTSUIPropertyTable mProperties;                            // +0x44
    uint32_t mSelectedRowColor = kBlack;                       // +0x68
    uint32_t mRowHeight = 0;                                   // +0x6c DEVIATION(init): 0x6e6742 leaves it as it was
    cRZAutoRefCount<cIGZUnknown> mFont;                        // +0x70
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;      // +0x74
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;         // +0x78
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;          // +0x7c
    cRZAutoRefCount<cIGZWinBtn> mAddButton;                    // +0x80
    cRZAutoRefCount<cIGZWinBtn> mRemoveButton;                 // +0x84
    cRZAutoRefCount<cIGZWinBtn> mNewGroupButton;               // +0x88
    cRZAutoRefCount<cIGZWinBtn> mDeleteGroupButton;            // +0x8c
    uint32_t mNaming = 0;                                      // +0x90: the name dialog was opened and not cancelled
    bool mShowing = false;                                     // +0x94
    bool mAskForName = false;                                  // +0x95: at the next tick, as there is no group yet
    uint32_t mState = kIdle;                                   // +0x98
    std::vector<Unidentified9C> mUnidentified9C;               // +0x9c
    uint32_t mSelected = 0;                                    // +0xa8: the neighbour selected in one of the two lists
    bool mSelectedIsCandidate = false;                         // +0xac: in the neighbour list, not the member list
    int32_t mFirstNewId = 1;                                   // +0xb0
    int32_t mNextId = 1;                                       // +0xb4
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                  // +0xb8
    cRZAutoRefCount<cTSWinProcGroupNameDialog> mNameDialog;    // +0xbc
    cRZAutoRefCount<cITSStringSet> mStrings;                   // +0xc0: the neighbourhood's, for the groups' names
    cRZString mCapacityFormat;                                 // +0xc4: from the calling tree
    int16_t mMaxMembers = 10;                                  // +0xe4
    std::vector<uint32_t> mCandidates;                         // +0xe8: person data ids
    std::map<uint32_t, NeighborRef> mNeighbors;                // +0xf4: by person data id
    std::vector<GroupRef> mGroups;                             // +0xfc
    TokensByName mSaved;                                       // +0x108: the groups there are; no token for a new one
    TokensByName mChanged;                                     // +0x110: the names SaveGroups has to look at
    uint32_t mCaller = 0;                                      // +0x118: the target's person data id

private:
    static constexpr uint32_t kBlack = 0xff000000;

    bool ReadCaller(cRZString *name);
    void SetHeading(uint32_t id, uint16_t format, const cRZString &name);
    void LoadStyle();
    void SetUpLists();
    bool AddRow(cITSWinListBox *list, uint32_t personDataId);
    void ShowGroups();
    void RemoveFromGroup(uint32_t personDataId);
    void MarkChanged(const cIGZString &name);
    bool ConfirmLeaving(bool othersStay);
    bool ConfirmDeleting();
    bool IsCallersGroup(cTSUIGroupInfo *group);
    bool CanWriteStrings();
    static TokenRef AddToken(cITSInventory *inventory, cTSUIGroupInfo *group, int16_t nameIndex);
    static void SaveMembers(cITSInventoryToken *token, const cTSUIGroupInfo::Members &members);
    void LoadGroup(cITSInventoryToken *token);
    uint32_t CellData() { return reinterpret_cast<uint32_t>(this); }
};

static_assert(sizeof(cTSWinProcManageGroups) == cTSWinProcManageGroups::kSize, "size");
static_assert(offsetof(cTSWinProcManageGroups, mGroup) == 0x14 && offsetof(cTSWinProcManageGroups, mTextColors) == 0x24 &&
                  offsetof(cTSWinProcManageGroups, mCanSelect) == 0x34 &&
                  offsetof(cTSWinProcManageGroups, mTarget) == 0x38 &&
                  offsetof(cTSWinProcManageGroups, mProperties) == 0x44 &&
                  offsetof(cTSWinProcManageGroups, mSelectedRowColor) == 0x68 &&
                  offsetof(cTSWinProcManageGroups, mFont) == 0x70 &&
                  offsetof(cTSWinProcManageGroups, mAddButton) == 0x80 &&
                  offsetof(cTSWinProcManageGroups, mNaming) == 0x90 &&
                  offsetof(cTSWinProcManageGroups, mAskForName) == 0x95 &&
                  offsetof(cTSWinProcManageGroups, mState) == 0x98 &&
                  offsetof(cTSWinProcManageGroups, mUnidentified9C) == 0x9c &&
                  offsetof(cTSWinProcManageGroups, mSelected) == 0xa8 &&
                  offsetof(cTSWinProcManageGroups, mFirstNewId) == 0xb0 &&
                  offsetof(cTSWinProcManageGroups, mWindow) == 0xb8 &&
                  offsetof(cTSWinProcManageGroups, mCapacityFormat) == 0xc4 &&
                  offsetof(cTSWinProcManageGroups, mMaxMembers) == 0xe4 &&
                  offsetof(cTSWinProcManageGroups, mCandidates) == 0xe8 &&
                  offsetof(cTSWinProcManageGroups, mNeighbors) == 0xf4 &&
                  offsetof(cTSWinProcManageGroups, mGroups) == 0xfc &&
                  offsetof(cTSWinProcManageGroups, mSaved) == 0x108 &&
                  offsetof(cTSWinProcManageGroups, mChanged) == 0x110 &&
                  offsetof(cTSWinProcManageGroups, mCaller) == 0x118,
              "layout");

extern "C" const uint8_t cTSWinProcManageGroups_Constructor; // 0x6e6742
extern "C" const uint8_t cTSWinProcManageGroups_Destructor;  // 0x6e6a53

extern "C" const OwnedVTable ts2_cTSWinProcManageGroups_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcManageGroups_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcManageGroups_object_vftable;
inline const void *cTSWinProcManageGroups::OwnVTable() { return &ts2_cTSWinProcManageGroups_vftable; }
inline const void *cTSWinProcManageGroups::OwnFaceVTable() { return &ts2_cTSWinProcManageGroups_face_vftable; }
inline const void *cTSWinProcManageGroups::OwnObjectVTable() { return &ts2_cTSWinProcManageGroups_object_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcManageGroupsSetPrice.cpp): each runs the member qualified; the calls inside
// stay virtual, as the original's.
struct cTSWinProcManageGroupsAdapters {
    using Self = cTSWinProcManageGroups;
    using Face = cITSObjectDialog;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, Window *window);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall AcceptGroups(Self *self);
    static bool __fastcall CancelGroups(Self *self);
    static void __fastcall SaveGroups(Self *self);
    static void __fastcall SetUpMemberList(Self *self);
    static bool __fastcall AddMemberRow(Self *self, void *, uint32_t personDataId);
    static void __fastcall UpdateCapacityText(Self *self);
    static bool __fastcall Show(cITSWinProcManageGroups *face);
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target);
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters);
    static void __fastcall Accept(Face *face);
    static cRZString *__fastcall GetName(Face *face);

    static void __fastcall OnGroupNamed(Self *self, void *, const cIGZString *name);
    static void __fastcall OnNamingCancelled(Self *self);
    static bool __fastcall LoadWindow(Self *self);
    static bool __fastcall CloseWindow(Self *self);
    static bool __fastcall SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out);
    static bool __fastcall Refill(Self *self);
    static bool __fastcall UpdateTitle(Self *self);
    static void __fastcall UpdateLists(Self *self, void *, bool groupsToo);
    static void __fastcall UpdateButtons(Self *self);
    static void __fastcall FillNeighborList(Self *self);
    static void __fastcall FillMemberList(Self *self);
    static void __fastcall FillGroupList(Self *self);
    static bool __fastcall AddNeighborRow(Self *self, void *, uint32_t personDataId);
    static void __fastcall SelectNeighbor(Self *self, void *, uint32_t personDataId, bool candidate);
    static void __fastcall SelectFirstMember(Self *self);
    static void __fastcall SelectFirstNeighbor(Self *self);
    static int32_t __fastcall GetGroupRowCount(Self *self);
    static bool __fastcall AddMember(Self *self);
    static bool __fastcall RemoveMember(Self *self);
    static bool __fastcall AskGroupName(Self *self);
    static bool __fastcall AskDeleteGroup(Self *self);
    static bool __fastcall DeleteGroup(Self *self);
    static void __fastcall PickCallersGroup(Self *self);
    static cTSUIGroupInfo *__fastcall FindGroupById(Self *self, void *, int32_t id);
    static cTSUIGroupInfo *__fastcall FindGroupByName(Self *self, void *, const cIGZString &name);
    static uint32_t __fastcall CountPlayable(Self *self, void *, cTSUIGroupInfo *group);
    static bool __fastcall HasSavedGroup(Self *self, void *, const cIGZString &name);
    static void __fastcall ClearGroups(Self *self);
    static void __fastcall ReserveIds(Self *self);
    static void __fastcall CommitIds(Self *self);
    static int16_t __fastcall FindFreeString(Self *self, void *, int16_t from, int16_t end);
    static void __fastcall LoadGroups(Self *self);
    static void __fastcall LoadNeighbors(Self *self);
    static bool __fastcall AddNeighbor(Self *self, void *, uint32_t personDataId, ifaces::cITSNeighborManager *neighbors,
                                       ifaces::GscObjectTable *objects, cITSNeighborhood *neighborhood,
                                       ifaces::cITSFamilyManager *families,
                                       const cTSWinProcManageGroups::FamilyIds *familyIds, bool candidate);
};
