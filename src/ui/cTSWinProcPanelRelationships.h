#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIBridgeRelationshipInfo.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcRelationshipDescription.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSWinProcRelationshipThumbnail;

// cITSWinProcPanelRelationships (iid 0x47e17d0f, 4 slots): the +0x164 face. Its one slot is the sub-panel's slot 10 again.
class cITSWinProcPanelRelationships : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x47e17d0f;

    virtual void SetWantsShown(uint32_t look) = 0;       // slot 3
};

// cTSWinProcPanelRelationships (0x198 bytes; class 0x47e17d0e; RVAs 1.18.0.187): the live mode panel with the selected
// Sim's relationships, a grid of cTSWinProcRelationshipThumbnail with buttons to show some of them only. A click on one
// opens a popup that describes it; a button opens the Sim's family tree.
//   +0x000 cRZWinProc4 (the game's vtable 0xde61ec, 46 slots)
//   +0x008 cITSWinProcGrid (0xde62a8, 4 slots)
//   +0x00c cIGZMessageTarget (0xde62bc, 4 slots)
//   +0x160 cITSWinProcUCPSubPanel (0xde62d0, 16 slots)
//   +0x164 cITSWinProcPanelRelationships (0xde6314, 4 slots)
class cTSWinProcPanelRelationships : public cTSWinProcGrid,
                                     public cITSWinProcUCPSubPanel,
                                     public cITSWinProcPanelRelationships {
public:
    static constexpr uint32_t kSize = 0x198;
    static constexpr uint32_t kClassId = 0x47e17d0e;
    static constexpr uint32_t kOriginalVTable = 0xde61ec;
    static constexpr uint32_t kOriginalGridVTable = 0xde62a8;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde62bc;
    static constexpr uint32_t kOriginalFaceVTable = 0xde62d0;
    static constexpr uint32_t kOriginalPanelVTable = 0xde6314;

    // Which relationships are shown.
    enum Filter : int32_t {
        kHousehold = 1,      // the Sims of the household
        kFamily = 2,
        kFriends = 3,        // and best friends, and those whose value ratio B is above nothing
        kLevels = 4,         // the levels of kind 1 above 4, highest level of kind 0 first; for teens and older humans
        kAll = 5,
    };
    enum Control : uint32_t {
        kLevelsButton = 0xba16775,
        kHouseholdButton = 0xba16776,
        kAllButton = 0xba16777,
        kFriendsButton = 0xba16778,
        kFamilyButton = 0xba16779,
        kFamilyTreeButton = 0xba1677f,
        // Of the family tree's script.
        kTreeWindow = 0x2000,
    };
    static constexpr uint32_t kCellScript = 0x49065005;
    static constexpr uint32_t kFamilyTreeScript = 0x49065190;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnPanelVTable();

    cTSWinProcPanelRelationships();                    // 0x65e3f4
    ~cTSWinProcPanelRelationships() noexcept override; // 0x65e5c0 (deleting: 0x65eaaa)
    cTSWinProcPanelRelationships(const cTSWinProcPanelRelationships &) = delete;
    cTSWinProcPanelRelationships &operator=(const cTSWinProcPanelRelationships &) = delete;

    static cITSWinProcPanelRelationships *__cdecl Create(); // 0x65ec5d: a new panel's +0x164 face
    static uint32_t __cdecl GetClassId();                   // 0x65eca0

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x65fb34
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x65ec21
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x660eb4: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x661649: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x661459

    // cTSWinProcGrid
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mRelationships.size()); } // slot 25 (folded 0x65ef9e)
    bool PopulateCell(GridCell *cell, uint32_t index) override;                        // slot 27, 0x6600a3
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;                 // slot 28, 0x65eb10
    void HideCell(GridCell *cell) override;                                            // slot 35, 0x65f3a4
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 39, 0x6613d6
    void OnSizeChanged() override;                                                     // slot 41, 0x661797

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel3() override {}
    void UnidentifiedPanel4() override;                            // slot 4, 0x65fc44: lists the relationships again
    void UnidentifiedPanel5() override { cTSWinProcPanelRelationships::UpdateLayout(); } // slot 5 (folded 0x660a04)
    RZUnknownSlot *SetFirst(void *object) override;                // slot 6 (folded 0x1f9ac0): who hears of a new size
    void SetShown(bool) override {}
    bool IsShown() override { return false; }
    void UnidentifiedPanel9(uint32_t) override {}
    void SetWantsShown(uint32_t look) override;                    // slot 10, 0x65fc62, and the +0x164 face's slot 3
    uint32_t UnidentifiedPanel11(uint32_t) override { return 0; }
    void UnidentifiedPanel12(uint32_t) override {}
    void UnidentifiedPanel13(cITSPerson *person) override;         // slot 13, 0x65fd1d: the selected Sim
    RZUnknownSlot *SetSecond(void *) override { return nullptr; }
    void *GetSecond() override { return nullptr; }

    void SetFilter(int32_t filter);                // 0x65f443: lists the relationships that pass, best first
    void ShowDescription(uint32_t personDataId);   // 0x660349: of the one with that Sim; hides the popup if it is not listed
    void HideDescription();                        // 0x65f318
    void ShowFamilyTree();                         // 0x660178

    nRZSTD::cNotificationHelp1 mWindowMessages;                               // +0x168
    int32_t mFilter = kAll;                                                   // +0x174
    std::vector<cRZAutoRefCount<cITSUIBridgeRelationshipInfo>> mRelationships; // +0x178
    // +0x184: not counted. DEVIATION(init): not set by 0x65e3f4
    cITSUIBridge *mBridge = nullptr;
    // +0x188: told when the panel's size changes; not counted. DEVIATION(init): not set by 0x65e3f4
    ifaces::cIGZWin *mSizeListener = nullptr;
    uint32_t mSelectedId = 0;                                                 // +0x18c: the described one's person data id
    bool mLevelsAvailable = true;                                             // +0x190: kLevels, for the selected Sim
    cRZAutoRefCount<cITSWinProcRelationshipDescription> mDescription;         // +0x194: made when first shown

private:
    bool PassesFilter(cITSUIBridgeRelationshipInfo *relationship) const;
    void ListRelationships();
    void UpdateFilterButtons(ifaces::cIGZWin *container);
    void PlaceDescription();
    // The thumbnail in a cell that is shown; null for a cell without one.
    static cRZAutoRefCount<cITSWinProcRelationshipThumbnail> ThumbnailOf(const GridCell &cell);
};
static_assert(sizeof(cTSWinProcPanelRelationships) == cTSWinProcPanelRelationships::kSize, "size");
static_assert(offsetof(cTSWinProcPanelRelationships, mWindowMessages) == 0x168, "layout");
static_assert(offsetof(cTSWinProcPanelRelationships, mFilter) == 0x174, "layout");
static_assert(offsetof(cTSWinProcPanelRelationships, mRelationships) == 0x178, "layout");
static_assert(offsetof(cTSWinProcPanelRelationships, mBridge) == 0x184, "layout");
static_assert(offsetof(cTSWinProcPanelRelationships, mSizeListener) == 0x188, "layout");
static_assert(offsetof(cTSWinProcPanelRelationships, mSelectedId) == 0x18c, "layout");
static_assert(offsetof(cTSWinProcPanelRelationships, mLevelsAvailable) == 0x190, "layout");
static_assert(offsetof(cTSWinProcPanelRelationships, mDescription) == 0x194, "layout");

// The orders of the list: whether `a` comes before `b`. A null comes before nothing.
struct RelationshipsByLevel { // 0x65e7fc: the higher level of kind 0
    bool operator()(cITSUIBridgeRelationshipInfo *a, cITSUIBridgeRelationshipInfo *b) const;
};
// 0x65e82a: the one the person's current, then their chosen interaction is with; those on the lot; the higher lifetime
// score; the catalog description; the first name.
struct RelationshipsByCloseness {
    cITSPerson *mPerson;
    bool operator()(cITSUIBridgeRelationshipInfo *a, cITSUIBridgeRelationshipInfo *b) const;
};

extern "C" const uint8_t cTSWinProcPanelRelationships_Constructor; // 0x65e3f4
extern "C" const uint8_t cTSWinProcPanelRelationships_Destructor;  // 0x65e5c0

extern "C" const OwnedVTable ts2_cTSWinProcPanelRelationships_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelRelationships_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelRelationships_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelRelationships_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelRelationships_panel_vftable;
inline const void *cTSWinProcPanelRelationships::OwnVTable() { return &ts2_cTSWinProcPanelRelationships_vftable; }
inline const void *cTSWinProcPanelRelationships::OwnGridVTable() { return &ts2_cTSWinProcPanelRelationships_grid_vftable; }
inline const void *cTSWinProcPanelRelationships::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcPanelRelationships_msgtarget_vftable;
}
inline const void *cTSWinProcPanelRelationships::OwnFaceVTable() { return &ts2_cTSWinProcPanelRelationships_face_vftable; }
inline const void *cTSWinProcPanelRelationships::OwnPanelVTable() { return &ts2_cTSWinProcPanelRelationships_panel_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPanelsPersonalityRelationships.cpp): each runs the member qualified.
struct cTSWinProcPanelRelationshipsAdapters {
    using Self = cTSWinProcPanelRelationships;
    using Info = cITSUIBridgeRelationshipInfo;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, Self::GridCell *cell);
    static void __fastcall HideCell(Self *self, void *, Self::GridCell *cell);
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static void __fastcall OnSizeChanged(Self *self);
    static void __fastcall UnidentifiedPanel4(cITSWinProcUCPSubPanel *face);
    static void __fastcall SetWantsShown(cITSWinProcUCPSubPanel *face, void *, uint32_t look);
    static void __fastcall UnidentifiedPanel13(cITSWinProcUCPSubPanel *face, void *, cITSPerson *person);
    static void __fastcall SetFilter(Self *self, void *, int32_t filter);
    static void __fastcall ShowDescription(Self *self, void *, uint32_t personDataId);
    static void __fastcall HideDescription(Self *self);
    static void __fastcall ShowFamilyTree(Self *self);
    static bool __fastcall ComesFirstByLevel(const RelationshipsByLevel *order, void *, Info *a, Info *b);
    static bool __fastcall ComesFirstByCloseness(const RelationshipsByCloseness *order, void *, Info *a, Info *b);
};
